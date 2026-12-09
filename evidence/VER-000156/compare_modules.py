"""Every module of the parts library, from the committed files and from the changed ones, twice each:
the same triangles? A module whose two runs of the SAME files differ is compared by volume, box and count."""
import collections, os, pathlib, struct, subprocess
root = pathlib.Path("tmp/stlexport")
os.environ["APPIMAGELAUNCHER_DISABLE"] = "1"
scad = "~/Applications/OpenSCAD-dev_c51a6e2ff9797feba3c1df7de0820dcb.AppImage"
mods = ["chassis", "belly_hatch", "dash", "hood", "kickstand_0", "kickstand_55", "knob_gear_r", "knob_gear_l", "pinion_r",
        "motor_cartridge_r", "motor_cartridge_l", "side_panel_l", "side_panel_r", "hinge_pins", "cyd_board", "modules_ref",
        "cables_ref", "toy", "bezel_rings", "badge", "hood_locks", "screen_bezel", "belt_trim", "feet", "chin_pads",
        "hood_felt_strips", "seam_line", "screen_image"]
out = root / "mods"; out.mkdir(exist_ok=True)
def facts(path):
    data = path.read_bytes(); n = struct.unpack_from("<I", data, 80)[0]
    t = collections.Counter(); vol = 0.0; lo = [1e9] * 3; hi = [-1e9] * 3
    for i in range(n):
        v = struct.unpack_from("<9f", data, 84 + 50 * i + 12); a, b, c = v[0:3], v[3:6], v[6:9]
        t[min((a, b, c), (b, c, a), (c, a, b))] += 1
        vol += (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6
        for k in range(9): lo[k % 3] = min(lo[k % 3], v[k]); hi[k % 3] = max(hi[k % 3], v[k])
    return t, n, vol, tuple(round(x, 4) for x in lo + hi)
exact = close = bad = 0
for m in mods:
    got = {}
    for tree in ("head", "work"):
        for run in (1, 2):
            target = out / f"{tree}-{m}-{run}.stl"
            r = subprocess.run([scad, str(root / tree / "hardware/cad_v2/probe.scad"), "-o", str(target), "--backend=Manifold",
                                "--export-format=binstl", "-D", f'which="{m}"'], capture_output=True, text=True)
            got[tree, run] = facts(target) if r.returncode == 0 and target.exists() else None
    if any(v is None for v in got.values()):
        bad += 1; print(f"FAILED    {m}"); continue
    h1, h2, w1, w2 = got["head", 1], got["head", 2], got["work", 1], got["work", 2]
    steady = h1[0] == h2[0] and w1[0] == w2[0]
    if h1[0] == w1[0]:
        exact += 1; print(f"IDENTICAL {m:20} {h1[1]:6} triangles, {h1[2] / 1000:9.3f} cm3")
    elif not steady and h1[1] == w1[1] and abs(h1[2] - w1[2]) < 0.01 and h1[3] == w1[3]:
        close += 1
        noise = sum((h1[0] - h2[0]).values()); diff = sum((h1[0] - w1[0]).values())
        print(f"SAME SIZE {m:20} {h1[1]:6} triangles, volume {h1[2] / 1000:9.3f} / {w1[2] / 1000:9.3f} cm3, same box; "
              f"triangles differing: {diff} committed-to-changed, {noise} between two runs of the committed files")
    else:
        bad += 1
        print(f"DIFFERENT {m:20} committed {h1[1]} tri {h1[2]:.3f} mm3 {h1[3]} | changed {w1[1]} tri {w1[2]:.3f} mm3 {w1[3]} | steady: {steady}")
print(f"{len(mods)} modules: {exact} identical triangle for triangle, {close} the same count, volume and box but not steady from run to run, {bad} different or failed")
