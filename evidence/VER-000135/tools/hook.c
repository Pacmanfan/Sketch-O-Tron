/* Scratch (REQ-CHAT-20261206-009): the device's stack along the host's call chains.
 * Built without -finstrument-functions and linked into an instrumented host binary (-O0, -no-pie).
 * Every function entered adds its weight (the frame the same function has in the firmware, 0 when the firmware
 * inlines it); while a root function is on the stack the deepest weighted chain is kept, with the device-only
 * depth below the top function (`leaf`: what it calls in the firmware that the host does not trace) added.
 * SOT_TRACE_WEIGHTS: "<hex addr> <frame> <leaf> <root 0|1> <name>" per line. SOT_TRACE_OUT: report file (append). */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NI __attribute__((no_instrument_function))
typedef struct { unsigned long addr; int frame, leaf, root; char* name; } Ent;
static Ent* tab; static size_t cap; static int loaded; static __thread int busy;
static pthread_t owner; static int haveOwner;
#define MAXD 8192
static __thread const Ent* stk[MAXD]; static __thread int sp; static __thread long sum;
static __thread int armed, rootAt; static __thread long base, best; static __thread const Ent* bestStk[MAXD]; static __thread int bestN; static __thread long bestLeaf;
static __thread long enters; static __thread int mute;
static Ent none = {0, 0, 0, 0, "?"};

NI static void load(void) {
    loaded = 1;
    const char* f = getenv("SOT_TRACE_WEIGHTS");
    if (!f) return;
    FILE* in = fopen(f, "r");
    if (!in) return;
    size_t n = 0; char line[8192];
    while (fgets(line, sizeof line, in)) n++;
    rewind(in);
    cap = 1; while (cap < n * 3) cap <<= 1;
    tab = calloc(cap, sizeof(Ent));
    while (fgets(line, sizeof line, in)) {
        Ent e; int used = 0;
        if (sscanf(line, "%lx %d %d %d %n", &e.addr, &e.frame, &e.leaf, &e.root, &used) < 4) continue;
        size_t l = strlen(line); if (l && line[l - 1] == '\n') line[l - 1] = 0;
        e.name = strdup(line + used);
        size_t i = (e.addr * 0x9E3779B97F4A7C15ul) >> 20 & (cap - 1);
        while (tab[i].addr) i = (i + 1) & (cap - 1);
        tab[i] = e;
    }
    fclose(in);
}
NI static const Ent* find(unsigned long a) {
    if (!tab) return &none;
    size_t i = (a * 0x9E3779B97F4A7C15ul) >> 20 & (cap - 1);
    while (tab[i].addr) { if (tab[i].addr == a) return &tab[i]; i = (i + 1) & (cap - 1); }
    return &none;
}
NI static void report(void) {
    const char* f = getenv("SOT_TRACE_OUT");
    FILE* out = f ? fopen(f, "a") : stderr;
    if (!out) return;
    const char* tag = getenv("SOT_TRACE_TAG");
    fprintf(out, "RUN %s: device stack below the root %ld bytes (frames %ld + device-only leaf %ld), %ld calls traced\n", tag ? tag : "", best, best - bestLeaf, bestLeaf, enters);
    long run = 0;
    for (int i = 0; i < bestN; i++) {
        if (bestStk[i]->frame == 0 && i + 1 < bestN) continue;
        run += bestStk[i]->frame;
        fprintf(out, "  %6d %6ld  %s\n", bestStk[i]->frame, run, bestStk[i]->name);
    }
    fprintf(out, "  %6ld %6ld  (device-only calls below the last function)\n", bestLeaf, run + bestLeaf);
    if (out != stderr) fclose(out);
}
NI void __cyg_profile_func_enter(void* fn, void* site) {
    (void)site;
    if (busy) return;
    busy = 1;
    if (!loaded) load();
    const Ent* e = find((unsigned long)fn);
    if (mute) { if (sp < MAXD) stk[sp] = &none; sp++; busy = 0; return; }
    if (sp < MAXD) stk[sp] = e;
    sp++;
    sum += e->frame;
    if (e->root == 2) mute = sp;
    if (!armed && e->root == 1) { armed = 1; rootAt = sp - 1; base = sum - e->frame; best = 0; bestN = 0; enters = 0; }
    if (armed) {
        enters++;
        long d = sum - base + e->leaf;
        if (d > best && sp <= MAXD) {
            best = d; bestLeaf = e->leaf; bestN = sp - rootAt;
            memcpy(bestStk, stk + rootAt, (size_t)bestN * sizeof(stk[0]));
        }
    }
    busy = 0;
}
NI void __cyg_profile_func_exit(void* fn, void* site) {
    (void)site; (void)fn;
    if (busy) return;
    busy = 1;
    if (sp > 0) {
        if (mute && sp == mute) mute = 0;
        sp--;
        if (sp < MAXD) {
            sum -= stk[sp]->frame;
            if (armed && sp == rootAt) { armed = 0; report(); }
        }
    }
    busy = 0;
}
