#!/usr/bin/env python3
"""Regenerate mfg/fm1_main from the saved KiCad project: checks, Gerbers, drills, BOM, placement, STEP, PDF.

    python3 tools/export_fab.py [--no-step]

Stops with nothing exported if ERC, DRC or schematic parity report anything.
"""
import concurrent.futures as cf, csv, json, math, os, shutil, subprocess, sys, zipfile
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "boards/fm1_main"; OUT = ROOT / "mfg/fm1_main"; G = OUT / "gerbers"
PCB, SCH = SRC / "fm1_main.kicad_pcb", SRC / "fm1_main.kicad_sch"
CLI = os.environ.get("BACKPLANE_KICAD_CLI") or shutil.which("kicad-cli") or sys.exit("kicad-cli not found")
LAYERS = "F.Cu,In1.Cu,In2.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts"

def cli(*a):
    r = subprocess.run([CLI, *map(str, a)], capture_output=True, text=True)
    if r.returncode: sys.exit(f"{' '.join(map(str, a[:4]))}: {r.stdout}{r.stderr}")

OUT.mkdir(parents=True, exist_ok=True); shutil.rmtree(G, ignore_errors=True); G.mkdir()
(OUT / "reports").mkdir(exist_ok=True)
erc, drc = OUT / "reports/erc.json", OUT / "reports/drc.json"
with cf.ThreadPoolExecutor() as ex:
    list(ex.map(lambda a: cli(*a), [
        ("sch", "erc", "--severity-all", "--format", "json", "-o", erc, SCH),
        ("pcb", "drc", "--severity-all", "--schematic-parity", "--format", "json", "-o", drc, PCB)]))
e, d = json.loads(erc.read_text()), json.loads(drc.read_text())
n = (sum(len(s["violations"]) for s in e["sheets"]), len(d["violations"]), len(d["unconnected_items"]), len(d["schematic_parity"]))
print("ERC %d, DRC %d, unconnected %d, parity %d" % n)
if any(n): sys.exit("not exported")

raw_bom, raw_pos = OUT / "reports/bom_raw.csv", OUT / "reports/positions_kicad.csv"
jobs = [
    ("pcb", "export", "gerbers", "-l", LAYERS, "--subtract-soldermask", "-o", str(G) + "/", PCB),
    ("pcb", "export", "drill", "--format", "excellon", "--excellon-units", "mm", "--excellon-separate-th",
     "--generate-map", "--map-format", "gerberx2", "-o", str(G) + "/", PCB),
    ("pcb", "export", "pos", "--format", "csv", "--units", "mm", "--side", "both", "--exclude-dnp", "-o", raw_pos, PCB),
    ("sch", "export", "bom", "--exclude-dnp", "--fields", "Reference,Value,Footprint,LCSC,MPN,Manufacturer,${QUANTITY}",
     "--labels", "Designator,Comment,Footprint,LCSC,MPN,Manufacturer,Qty", "--group-by", "Value,Footprint,LCSC,MPN",
     "--ref-range-delimiter", "", "-o", raw_bom, SCH),
    ("sch", "export", "pdf", "-o", OUT / "fm1_main_schematic.pdf", SCH)]
if "--no-step" not in sys.argv:
    jobs.append(("pcb", "export", "step", "--force", "--subst-models", "--no-dnp", "--user-origin", "50x50mm", "-o", OUT / "fm1_main.step", PCB))
with cf.ThreadPoolExecutor() as ex: list(ex.map(lambda a: cli(*a), jobs))

# BOM: one line per orderable part (the key switches differ only in their note name)
snap = json.loads((ROOT / "tools/stock_snapshot.json").read_text())["parts"]; lines = {}
for r in csv.DictReader(raw_bom.open()):
    if not r["LCSC"] or not r["MPN"]: sys.exit(f"{r['Designator']}: no part number")
    l = lines.setdefault(r["LCSC"], {**r, "Designator": []}); l["Designator"] += r["Designator"].split(",")
    if r["Comment"] != l["Comment"]: l["Comment"] = r["MPN"]
total = 0; placed = set()
with (OUT / "fm1_main_bom.csv").open("w", newline="") as f:
    w = csv.writer(f); w.writerow(["Comment", "Designator", "Footprint", "LCSC", "MPN", "Manufacturer", "Qty", "Unit USD", "Line USD", "Stock 2026-12-22"])
    for l in sorted(lines.values(), key=lambda l: l["Designator"][0]):
        q = len(l["Designator"]); s = snap[l["LCSC"]]; total += q * s["price_usd_1"]; placed |= set(l["Designator"])
        w.writerow([l["Comment"], ",".join(l["Designator"]), l["Footprint"].split(":")[1], l["LCSC"], l["MPN"], l["Manufacturer"], q, s["price_usd_1"], round(q * s["price_usd_1"], 4), s["stock"]])

# Placement: rotation and origin of the fab's own library footprints
cor = json.loads((ROOT / "tools/placement_corrections.json").read_text())["parts"]
part = {r: l["LCSC"] for l in lines.values() for r in l["Designator"]}; seen = set()
with (OUT / "fm1_main_cpl.csv").open("w", newline="") as f:
    w = csv.writer(f); w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
    for r in csv.DictReader(raw_pos.open()):
        if r["Ref"] not in part: sys.exit(f"{r['Ref']} is placed but not in the BOM")
        c = cor.get(part[r["Ref"]], {"rot": 0, "dx": 0, "dy": 0}); k = float(r["Rot"]); a = math.radians(k)
        x = float(r["PosX"]) + c["dx"] * math.cos(a) + c["dy"] * math.sin(a)
        y = float(r["PosY"]) - (-c["dx"] * math.sin(a) + c["dy"] * math.cos(a))
        w.writerow([r["Ref"], f"{x:.4f}", f"{y:.4f}", {"top": "T", "bottom": "B"}[r["Side"]], f"{(k + c['rot']) % 360:g}"]); seen.add(r["Ref"])
if seen != placed: sys.exit(f"BOM and placement differ: {seen ^ placed}")

with zipfile.ZipFile(OUT / "fm1_main_gerbers.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for p in sorted(G.iterdir()):
        if "-drl_map" not in p.name: z.write(p, p.name)
print(f"{len(lines)} BOM lines, {len(placed)} parts placed, USD {total:.2f} per board at quantity-1 prices")
print("lowest stock:", sorted((snap[l]["stock"], lines[l]["MPN"]) for l in lines)[:5])
