"""Made-up drives with a known price per corner: the report has to find it back."""
import os, random, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools"))
import trip_report as t
rnd = random.Random(4)
def drive(a, b, noise, **k):
    e, c, oc = rnd.uniform(60, 400), rnd.uniform(1, 14), rnd.uniform(1, 14)
    r = dict(date="", result="arrived", route=rnd.choice(["mod", "game"]), corners=c, sharp=0, length_m=e * 15, highway_m=0, estimate_s=e, other_corners=oc, other_length_m=e * 15,
             other_highway_m=0, other_estimate_s=e, standing_s=7, on_foot_s=0, driven_m=e * 15, top_kmh=100, reroutes=0, wanted=0, left_m=9, corner_metres=1250, prefer_highways=2)
    r["time_s"] = a * e + b * c + 7 + rnd.gauss(0, noise); r.update(k); return r
a, b, ea, eb = t.fit([drive(0.8, 6, 0) for _ in range(5)]); assert abs(a - .8) < 1e-6 and abs(b - 6) < 1e-6
hits = 0
for _ in range(200):
    a, b, ea, eb = t.fit([drive(0.8, 6, 12) for _ in range(40)]); hits += abs(b - 6) < 2 * eb
assert hits >= 180, hits                            # the margin has to be honest: 95% of the time
bad = [drive(5, 90, 0, result="cancelled"), drive(5, 90, 0, wanted=2), drive(5, 90, 0, on_foot_s=40), drive(5, 90, 0, driven_m=99999)]
text = t.report([drive(0.8, 6, 3) for _ in range(40)] + bad); assert "44 drives, 40 usable" in text and "a corner costs 6." in text or "a corner costs 5." in text, text
assert "Too few" in t.report([]) and "Too few" in t.report([drive(1, 1, 0)]); print(text); print("trip report: all checks passed")
