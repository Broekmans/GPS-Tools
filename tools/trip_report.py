#!/usr/bin/env python3
"""What a corner really costs, from the drives in GpsTools-trips.csv.   trip_report.py <file.csv>

Fits   driving time = A x the game's estimate + B x corners   to the drives that followed their route.
A: how your speed compares to the game's estimate. B: seconds lost per corner.
Only reads the file; it changes no settings."""
import csv, math, sys

UNITS_PER_METRE, UNITS_PER_SECOND = 11, 150      # the game's price of a metre in town, and of a second


def load(path):
    with open(path, newline="") as f:
        rows = []
        for r in csv.DictReader(f):
            try:
                rows.append({k: v if k in ("date", "result", "route") else float(v) for k, v in r.items()})
            except (TypeError, ValueError):
                pass                                # a line cut off by a crash
        return rows


def why_not(r):
    if r["result"] != "arrived": return "not driven to the end"
    if r["on_foot_s"] > 5: return "partly on foot"
    if r["wanted"] > 0: return "police chase"
    if not 0.8 <= r["driven_m"] / max(r["length_m"], 1) <= 1.25: return "did not follow the route"
    if r["estimate_s"] <= 0 or r["time_s"] <= r["standing_s"]: return "no usable times"
    return None


def fit(rows):
    """Least squares for time = A*estimate + B*corners; each drive weighs by 1/estimate, as long drives vary more."""
    pts = [(r["estimate_s"], r["corners"], r["time_s"] - r["standing_s"] - r["on_foot_s"], 1 / r["estimate_s"]) for r in rows]
    ee, ec, cc, et, ct = (sum(w * f(e, c, t) for e, c, t, w in pts) for f in
                          (lambda e, c, t: e * e, lambda e, c, t: e * c, lambda e, c, t: c * c, lambda e, c, t: e * t, lambda e, c, t: c * t))
    det = ee * cc - ec * ec
    if len(pts) < 3 or det <= 1e-6 * ee * cc: return None
    a, b = (cc * et - ec * ct) / det, (ee * ct - ec * et) / det
    var = sum(w * (t - a * e - b * c) ** 2 for e, c, t, w in pts) / (len(pts) - 2)
    return a, b, math.sqrt(var * cc / det), math.sqrt(var * ee / det)


def report(rows):
    out, good, skipped = [], [], {}
    for r in rows:
        w = why_not(r)
        if w: skipped[w] = skipped.get(w, 0) + 1
        else: good.append(r)
    out.append(f"{len(rows)} drives, {len(good)} usable" + "".join(f"\n  left out, {k}: {n}" for k, n in sorted(skipped.items())))
    for kind, name in (("mod", "GPS Tools"), ("game", "Game's route"), ("detour", "Via a marker"), ("same", "Both the same")):
        g = [r for r in good if r["route"] == kind]
        if g:
            t, e, s, c = (sum(r[k] for r in g) for k in ("time_s", "estimate_s", "standing_s", "corners"))
            out.append(f"{name:14} {len(g):3} drives, {c / len(g):.1f} corners on average, real time {t / e:.2f} x the estimate, {100 * s / t:.0f}% standing still")
    f = fit(good)
    if not f:
        out.append("Too few different drives to say what a corner costs.")
        return "\n".join(out)
    a, b, ea, eb = f
    out.append(f"Your speed: {a:.2f} x the estimated time (+/- {2 * ea:.2f}); a corner costs {b:.1f} s (+/- {2 * eb:.1f})")
    if len(good) < 20 or b < 2 * eb: out.append("Not certain yet: more drives are needed, about half of them with the mod off.")
    if a > 0 and b > 0:
        out.append(f"In time, a corner is worth {b / a * UNITS_PER_SECOND / UNITS_PER_METRE:.0f} m of town road; 'Extra metres per corner' is the setting for that.")
        d = [a * (r["other_estimate_s"] - r["estimate_s"]) + b * (r["other_corners"] - r["corners"]) for r in good if r["route"] in ("mod", "game")]
        d = [x if r["route"] == "mod" else -x for x, r in zip(d, [r for r in good if r["route"] in ("mod", "game")])]
        if d:
            m = sum(d) / len(d)
            out.append(f"By this fit the mod's route is on average {abs(m):.0f} s {'faster' if m >= 0 else 'slower'} than the game's, over {len(d)} drives.")
    return "\n".join(out)


if __name__ == "__main__":
    if len(sys.argv) != 2: sys.exit(__doc__)
    print(report(load(sys.argv[1])))
