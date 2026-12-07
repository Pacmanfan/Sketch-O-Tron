#!/usr/bin/env python3
"""Worst-case stack depth of a call tree in the firmware, from its ELF (scratch tool, REQ-CHAT-20261206-009).

The firmware is built for the Xtensa windowed ABI: every compiled function starts with `entry a1, N`, which is its
whole frame (locals, outgoing arguments and the register save areas), so the frame of every function in the image,
the IDF's and the libraries' included, is read from the disassembly; direct calls are `call4/8/12 <target>`.
Indirect calls (`callx*`: virtual functions, std::function, C tables) have no target in the image: they are listed
for the chain that is asked about, and resolved by hand in a map file (`caller-substring -> callee-substring`,
one per line, tab-separated; several lines for one caller add several callees).

  stackgraph.py <disassembly> <root-substring> [--map FILE] [--top N] [--stop SUBSTR ...]

Prints the deepest chain below the root with each frame, the indirect call sites met on it that the map does not
resolve, and the calls into the ROM (no body in the image).
"""
import re
import sys
from collections import defaultdict

SYM = re.compile(r"^([0-9a-f]{8}) <(.*)>:$")
INS = re.compile(r"^([0-9a-f]{8}):\t[0-9a-f]+\s+\t?(\S+)\t?(.*)$")
TGT = re.compile(r"^([0-9a-f]+) <(.*)>$")
LIT = re.compile(r"\(([0-9a-f]{8}) <[^>]*>?")


class Fn:
    __slots__ = ("addr", "name", "frame", "calls", "indirect", "jumps", "movsp", "size")

    def __init__(self, addr, name):
        self.addr, self.name, self.frame = addr, name, 0
        self.calls = set()      # addresses called directly
        self.indirect = 0       # callx sites
        self.jumps = set()      # addresses jumped to outside this symbol
        self.movsp = 0          # dynamic stack adjustments (alloca / VLA)
        self.size = 0


def parse(path):
    fns, cur, order = {}, None, []
    lit, count = {}, 0
    with open(path, errors="replace") as f:
        for line in f:
            line = line.rstrip("\n")
            m = SYM.match(line)
            if m:
                lit = {}
                cur = Fn(int(m.group(1), 16), m.group(2))
                # several names at one address: keep the first
                if cur.addr not in fns:
                    fns[cur.addr] = cur
                    order.append(cur)
                else:
                    cur = fns[cur.addr]
                continue
            if cur is None:
                continue
            m = INS.match(line)
            if not m:
                continue
            op, args = m.group(2), m.group(3).strip()
            cur.size = int(m.group(1), 16) - cur.addr
            count += 1
            if op == "l32r":
                reg = args.split(",")[0].strip()
                t = LIT.search(args)
                if t and int(t.group(1), 16) >= 0x40000000:
                    lit[reg] = (int(t.group(1), 16), count)
                else:
                    lit.pop(reg, None)
            elif op not in ("callx0", "callx4", "callx8", "callx12") and args:
                first = args.split(",")[0].strip()
                if first in lit and op not in ("s32i", "s32i.n", "s16i", "s8i", "beqz", "bnez", "beqz.n", "bnez.n", "memw") and not op.startswith("b"):
                    lit.pop(first, None)
            if op == "entry":
                n = args.split(",")[-1].strip()
                cur.frame = int(n, 0)
            elif op in ("call0", "call4", "call8", "call12"):
                t = TGT.match(args)
                if t:
                    cur.calls.add(int(t.group(1), 16))
            elif op in ("callx0", "callx4", "callx8", "callx12"):
                # -mlongcalls: a call is `l32r aN, <literal>` (the literal is the callee's address, which the
                # disassembler names) and `callx8 aN`; without such a load just before, the call is indirect.
                reg = args.strip()
                hit = lit.get(reg)
                if hit and count - hit[1] <= 12:
                    cur.calls.add(hit[0])
                else:
                    cur.indirect += 1
            elif op in ("j", "j.l") or (op.startswith("b") and "<" in args):
                t = TGT.match(args.split(",")[-1].strip())
                if t:
                    cur.jumps.add(int(t.group(1), 16))
            elif op == "movsp":
                cur.movsp += 1
    return fns, order


def main():
    args = sys.argv[1:]
    dis, root = args[0], args[1]
    mapfile, top, stops = None, 1, []
    drop = ["__assert_func", "abort", "esp_system_abort", "panic_abort", "__stack_chk_fail", "_esp_error_check_failed",
            "__cxa_throw", "std::__throw_", "esp_log_write", "esp_log_writev", "esp_rom_printf", "log_printf", "esp_restart",
            "__cxa_allocate_exception", "std::terminate", "__cxa_bad_", "esp_log_timestamp", "_Unwind_Resume", "__cxa_rethrow",
            "esp_log", "__sinit", "lock_init_generic"]
    sites = None
    i = 2
    while i < len(args):
        if args[i] == "--map":
            mapfile = args[i + 1]; i += 2
        elif args[i] == "--top":
            top = int(args[i + 1]); i += 2
        elif args[i] == "--stop":
            stops.append(args[i + 1]); i += 2
        elif args[i] == "--drop":
            drop.append(args[i + 1]); i += 2
        elif args[i] == "--keep":
            drop = [d for d in drop if d != args[i + 1]]; i += 2
        elif args[i] == "--sites":
            sites = args[i + 1]; i += 2
        else:
            i += 1
    fns, order = parse(dis)
    starts = sorted(fns)
    import bisect

    def owner(addr):
        k = bisect.bisect_right(starts, addr) - 1
        return fns[starts[k]] if k >= 0 else None

    def find(sub, exact=False):
        hits = [f for f in order if (f.name == sub if exact else sub in f.name)]
        return hits

    extra = defaultdict(set)
    unresolved_ok = set()
    if mapfile:
        for line in open(mapfile):
            line = line.rstrip("\n")
            if not line or line.startswith("#"):
                continue
            a, b = line.split("\t")[:2]
            callers = find(a[1:], True) if a.startswith("=") else find(a)
            if b == "-":      # the caller's indirect calls are known to be shallow / not on the chain
                for c in callers:
                    unresolved_ok.add(c.addr)
                continue
            callees = find(b[1:], True) if b.startswith("=") else find(b)
            if not callers or not callees:
                print("map: no match for %r -> %r (%d, %d)" % (a, b, len(callers), len(callees)), file=sys.stderr)
            for c in callers:
                for d in callees:
                    extra[c.addr].add(d.addr)
                unresolved_ok.add(c.addr)

    memo, onstack = {}, set()
    cycles = []

    def dropped(g):
        return any(g.name == d or g.name.startswith(d) for d in drop)

    def edges(f):
        out = set()
        for a in f.calls:
            g = fns.get(a) or owner(a)
            if g is not None and (g.addr == a or g.frame == 0):
                out.add(g.addr)
            elif g is not None:
                out.add(g.addr)
        for a in f.jumps:
            g = owner(a)
            if g is not None and g.addr != f.addr and a == g.addr:
                out.add(g.addr)   # a jump to another symbol's start: a tail part (.cold / .part) or an asm continuation
        out |= extra.get(f.addr, set())
        return {a for a in out if not dropped(fns[a])}

    def depth(addr):
        if addr in memo:
            return memo[addr]
        f = fns[addr]
        if any(s in f.name for s in stops):
            memo[addr] = (f.frame, None)
            return memo[addr]
        if addr in onstack:
            cycles.append(f.name)
            return (0, None)
        onstack.add(addr)
        best, via = 0, None
        for e in sorted(edges(f)):
            d, _ = depth(e)
            if d > best:
                best, via = d, e
        onstack.discard(addr)
        memo[addr] = (f.frame + best, via)
        return memo[addr]

    sys.setrecursionlimit(100000)
    roots = find(root[1:], True) if root.startswith("=") else find(root)
    if not roots:
        print("no function matches", root); return 1
    for r in roots[:top if top > 1 else len(roots)]:
        total, _ = depth(r.addr)
        print("== %s: %d bytes" % (r.name, total))
        a, run = r.addr, 0
        while a is not None:
            f = fns[a]
            run += f.frame
            d, via = memo.get(a, (f.frame, None))
            notes = []
            if f.indirect and a not in unresolved_ok:
                notes.append("%d indirect call(s) not mapped" % f.indirect)
            if f.movsp:
                notes.append("dynamic stack (movsp x%d)" % f.movsp)
            if f.size == 0 and f.frame == 0:
                notes.append("no body here")
            print("  %6d  %6d  %s%s" % (f.frame, run, f.name[:150], ("   [" + "; ".join(notes) + "]") if notes else ""))
            a = via
    if cycles:
        print("cycles met (counted once): " + ", ".join(sorted(set(cycles))[:20]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
