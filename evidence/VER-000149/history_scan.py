#!/usr/bin/env python3
"""Has a commit of one request ever carried a manifest row of another request?

Read-only. For every commit that touches work/work.txt, evidence/evidence.txt
or docs/decisions/decisions.txt, each row the commit adds or changes is traced
to the request that owns it (work record -> **Request:**; evidence row -> its
work -> request; decision record -> **Request:**) and compared with the
request(s) the commit names (Request-Id trailers, else REQ ids in its message).

Usage: python3 history_scan.py [<repository>]
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
MANIFESTS = ["work/work.txt", "evidence/evidence.txt", "docs/decisions/decisions.txt"]
REQ = re.compile(r"REQ-[A-Z]+-\d{8}-\d{3}")


def git(*args):
    return subprocess.run(["git", *args], cwd=str(ROOT), capture_output=True, text=True, check=True).stdout


def request_in(text):
    """The request a record names in its **Request:** header."""
    m = re.search(r"^\*\*Request:\*\*\s*(.+)$", text, re.MULTILINE)
    if not m:
        return None
    line = m.group(1)
    ids = REQ.findall(line) or [x.upper() for x in re.findall(r"req-[a-z]+-\d{8}-\d{3}", line)]
    return ids[0] if ids else None


WORK_REQUEST, ADR_REQUEST = {}, {}
for f in (ROOT / "work").glob("*/WORK-*.md"):
    WORK_REQUEST[f.name[:11]] = request_in(f.read_text(encoding="utf-8"))
for f in (ROOT / "docs/decisions").glob("ADR-*.md"):
    ADR_REQUEST[f.name[:10]] = request_in(f.read_text(encoding="utf-8"))


def owner(row):
    rid = row.split("|")[0].strip()
    if rid.startswith("WORK-"):
        return rid, WORK_REQUEST.get(rid)
    if rid.startswith("VER-"):
        works = re.findall(r"WORK-\d{6}", row)
        return rid, (WORK_REQUEST.get(works[0]) if works else None)
    if rid.startswith("ADR-"):
        return rid, ADR_REQUEST.get(rid)
    return rid, None


commits = git("log", "--format=%H", "--", *MANIFESTS).split()
rows = unknown = 0
found = []
for c in commits:
    message = git("log", "-1", "--format=%B", c)
    named = set(re.findall(r"^Request-Id:\s*(\S+)", message, re.MULTILINE)) or set(REQ.findall(message))
    for line in git("show", "--format=", "--unified=0", c, "--", *MANIFESTS).splitlines():
        if not line.startswith("+") or line.startswith("+++") or not re.match(r"\+(WORK|VER|ADR)-\d{6} \|", line):
            continue
        rows += 1
        rid, req = owner(line[1:])
        if req is None or not named:
            unknown += 1
            continue
        if req not in named:
            found.append((c[:7], git("log", "-1", "--format=%ad", "--date=iso", c).strip(), sorted(named), rid, req))

print(f"commits that touch a manifest: {len(commits)}")
print(f"rows added or changed in them: {rows}; not traceable to a request (no Request: header, or a commit that names none): {unknown}")
print(f"rows committed under a request that does not own them: {len(found)}")
for c, when, named, rid, req in found:
    print(f"  {c} {when}  commit of {', '.join(named)}  carries {rid}, which belongs to {req}")
