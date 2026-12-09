"""The hood from the committed and from the changed library, six runs each: which triangle sets and vertex sets occur?"""
import collections, hashlib, os, pathlib, struct, subprocess
root = pathlib.Path("tmp/stlexport")
os.environ["APPIMAGELAUNCHER_DISABLE"] = "1"
scad = "~/Applications/OpenSCAD-dev_c51a6e2ff9797feba3c1df7de0820dcb.AppImage"
out = root / "hood"; out.mkdir(exist_ok=True)
def read(path):
    data = path.read_bytes(); n = struct.unpack_from("<I", data, 80)[0]
    tris = collections.Counter(); verts = set()
    for i in range(n):
        v = struct.unpack_from("<9f", data, 84 + 50 * i + 12); a, b, c = v[0:3], v[3:6], v[6:9]
        tris[min((a, b, c), (b, c, a), (c, a, b))] += 1; verts.update((a, b, c))
    return tris, verts
seen = {}
sets = {}
for tree in ("head", "work"):
    for run in range(1, 7):
        target = out / f"{tree}-{run}.stl"
        subprocess.run([scad, str(root / tree / "hardware/cad_v2/probe.scad"), "-o", str(target), "--backend=Manifold",
                        "--export-format=binstl", "-D", 'which="hood"'], capture_output=True, text=True)
        tris, verts = read(target)
        key = hashlib.sha256(repr(sorted(tris.items())).encode()).hexdigest()[:8]
        vkey = hashlib.sha256(repr(sorted(verts)).encode()).hexdigest()[:8]
        seen.setdefault(tree, []).append((key, vkey)); sets[key] = (tris, verts)
for tree, rows in seen.items():
    print(tree, "triangle sets:", " ".join(k for k, _ in rows), "| vertex sets:", " ".join(v for _, v in rows))
keys = list(sets)
for i in range(len(keys)):
    for j in range(i + 1, len(keys)):
        a, b = sets[keys[i]], sets[keys[j]]
        only = sum((a[0] - b[0]).values())
        va = a[1] - b[1]; vb = b[1] - a[1]
        far = 0.0
        for p in list(va)[:400]:
            far = max(far, min(sum((p[k] - q[k]) ** 2 for k in range(3)) for q in b[1]) ** 0.5)
        print(f"{keys[i]} against {keys[j]}: {only} triangles only in one; vertices only in one: {len(va)} / {len(vb)}; the farthest of them is {far:.6f} mm from a vertex of the other")
