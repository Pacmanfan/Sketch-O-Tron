#!/usr/bin/env python3
"""weights.py <device disassembly> <host binary> <out> [--alias 'host skeleton=bytes' ...] [--root SKEL]
Scratch (REQ-CHAT-20261206-009): for every function of the instrumented host binary, the frame the same function has
in the firmware (matched by name without argument and template lists), and the device-only depth below it (what it
calls directly in the firmware that the host binary has no function for: libm, libgcc, the heap, clones)."""
import re, subprocess, sys
sys.path.insert(0, "."); sys.setrecursionlimit(100000)
import stackgraph

def skel(n):
    n = re.sub(r"\[clone [^\]]*\]", "", n).replace("[abi:cxx11]", "")
    n = n.replace("(anonymous namespace)", "@anon@").replace("operator()", "operator@call@")
    for op in ("operator<<=", "operator>>=", "operator<<", "operator>>", "operator<=", "operator>=", "operator->", "operator<", "operator>"):
        n = n.replace(op, "operator@" + str(abs(hash(op)) % 997) + "@")
    for o, c in (("<", ">"), ("(", ")")):
        prev = None
        while prev != n:
            prev = n
            n = re.sub(re.escape(o) + r"[^" + re.escape(o) + re.escape(c) + r"]*" + re.escape(c), "\x01" if o == "(" else "", n)
    n = n.replace("\x01", "()").replace(" const", "").strip()
    parts = n.split(" ")
    return parts[-1] if parts else n

def canon(n):
    """the full name with the integer types that differ between the 64-bit host and the 32-bit device made one"""
    n = re.sub(r"\[clone [^\]]*\]", "", n).replace("[abi:cxx11]", "").strip()
    n = re.sub(r"\b(unsigned long long|long long|unsigned long|unsigned int|long|int|unsigned)\b", "I", n)
    n = re.sub(r"\b(\d+)(ul|u|l|ull|ll)\b", r"\1", n)
    return re.sub(r"\s+", " ", n)

def demangle(names):
    out = subprocess.run(["c++filt"], input="\n".join(names), capture_output=True, text=True).stdout.split("\n")
    return out[:len(names)]

args = sys.argv[1:]
dis, host, outp = args[0], args[1], args[2]
alias, roots = {}, []
i = 3
while i < len(args):
    if args[i] == "--alias": k, v = args[i + 1].rsplit("=", 1); alias[k] = int(v); i += 2
    elif args[i] == "--root": roots.append(args[i + 1]); i += 2
    else: i += 1
fns, order = stackgraph.parse(dis)
# device names: demangle the clones the disassembler left mangled ("_Z...$constprop$0")
raw = [f.name for f in order]
base = [re.sub(r"\$(constprop|isra|part|cold|lto_priv)(\$\d+)?", "", n) for n in raw]
dem = demangle(base)
dskel, SK, CL, dcan = {}, {}, {}, {}
for f, n, r in zip(order, dem, raw):
    SK[f.addr] = skel(n); CL[f.addr] = "$" in r or "[clone" in r
    dskel.setdefault(SK[f.addr], []).append(f)
    dcan.setdefault(canon(n), []).append(f)
nm = subprocess.run(["nm", "-C", "--defined-only", host], capture_output=True, text=True).stdout.split("\n")
hostsk = {}
hostfns = []
for line in nm:
    m = re.match(r"^([0-9a-f]+) [TtWw] (.*)$", line)
    if not m: continue
    s = skel(m.group(2)); hostfns.append((int(m.group(1), 16), m.group(2), s)); hostsk[s] = 1
drop = ["__assert_func", "abort", "esp_system_abort", "panic_abort", "__stack_chk_fail", "_esp_error_check_failed", "__cxa_throw", "std::__throw_",
        "esp_log", "esp_rom_printf", "log_printf", "esp_restart", "__cxa_allocate_exception", "std::terminate", "__cxa_bad_", "_Unwind_Resume",
        "__cxa_rethrow", "__sinit", "lock_init_generic", "__cxa_guard", "__cxa_end_catch", "__cxa_begin_catch", "__gxx_personality"]
import bisect
starts = sorted(fns)
def owner(a):
    k = bisect.bisect_right(starts, a) - 1
    return fns[starts[k]] if k >= 0 else None
memo = {}
def only(f, seen=()):
    """device-only depth below f: callees the host has no function for"""
    if f.addr in memo: return memo[f.addr]
    if f.addr in seen: return 0
    best = 0
    tg = set(f.calls) | {a for a in f.jumps if owner(a) is not None and owner(a).addr == a and a != f.addr}
    for a in tg:
        g = fns.get(a) or owner(a)
        if g is None or g.addr == f.addr: continue
        if any(g.name.startswith(d) for d in drop): continue
        if SK[g.addr] in hostsk and not CL[g.addr]: continue     # traced on the host when it is called
        best = max(best, g.frame + only(g, seen + (f.addr,)))
    memo[f.addr] = best
    return best
n = 0
with open(outp, "w") as out:
    for addr, name, s in hostfns:
        frame = leaf = 0
        c = canon(name)
        if s in alias:
            frame = alias[s]
        elif c in dcan or s in dskel:
            cands = dcan[c] if c in dcan else dskel[s]
            if c not in dcan and len({x.frame for x in cands}) > 1: name = "(*) " + name   # several candidates: the largest
            frame = max(c.frame for c in cands)
            leaf = max(only(c) for c in cands)
            n += 1
        # root column: 1 = a root, 2 = an alias: the figure stands for everything below it on the device, so what
        # the host's own stand-in calls is not counted
        out.write("%x %d %d %d %s\n" % (addr, frame, leaf, 1 if s in roots else (2 if s in alias else 0), name[:300]))
print("host functions %d, matched to the firmware %d" % (len(hostfns), n))
