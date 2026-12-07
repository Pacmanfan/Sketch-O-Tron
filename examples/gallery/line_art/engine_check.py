"""Checks of a finished route that need nothing but Python (make_line_art.py --check)."""
import math


def revisited(route, near=0.35, gap=4.0, step=0.25, run=3.0):
    """Length of the route that goes back over an earlier part of itself: where it stays
    within `near` units of line drawn more than `gap` units of line earlier for at least
    `run` units on end. A crossing is over in a unit or so and is not counted; going back
    along a line is counted for the whole way back. A single stroke that never retraces
    keeps this to a few percent of its length (lines that cross at a very flat angle)."""
    first = {}
    lag = int(gap / step)
    samples = []
    carry = 0.0
    for (ax, ay), (bx, by) in zip(route[:-1], route[1:]):
        seg = math.hypot(bx - ax, by - ay)
        if seg <= 0:
            continue
        t = carry
        while t < seg:
            u = t / seg
            samples.append((ax + (bx - ax) * u, ay + (by - ay) * u))
            t += step
        carry = t - seg
    r2 = near * near
    need = int(run / step)
    total = streak = 0
    for i, (x, y) in enumerate(samples):
        j = i - lag
        if j >= 0:
            px, py = samples[j]
            first.setdefault((int(px // near), int(py // near)), j)
        gx, gy = int(x // near), int(y // near)
        found = False
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                k = first.get((gx + dx, gy + dy))
                if k is not None and (x - samples[k][0]) ** 2 + (y - samples[k][1]) ** 2 <= r2:
                    found = True
                    break
            if found:
                break
        if found:
            streak += 1
        else:
            if streak >= need:
                total += streak
            streak = 0
    if streak >= need:
        total += streak
    return total * step
