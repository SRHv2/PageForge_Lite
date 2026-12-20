#!/usr/bin/env python3
"""Part 5: build report/report.html (and report/PageForge_Lite_Report.pdf).

Fills the results table in report/report.src.html from results/results.csv, so
the report always shows the numbers the experiments produced. If Google Chrome
is installed, it also prints the page to PDF.

Usage: python3 scripts/build_report.py [--team "names"]
"""
import csv
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "report", "report.src.html")
HTML = os.path.join(ROOT, "report", "report.html")
PDF = os.path.join(ROOT, "report", "PageForge_Lite_Report.pdf")
CSV = os.path.join(ROOT, "results", "results.csv")
LABEL = {"lru": "LRU", "clock": "Clock", "lru2": "LRU-2", "arc": "ARC"}
INDEX = {"-": "", "hash": " hash", "btree": " B+tree"}

team = "[names and registration numbers]"
if "--team" in sys.argv:
    team = sys.argv[sys.argv.index("--team") + 1]

rows = list(csv.DictReader(open(CSV)))


def table(subset, caption):
    best = {}
    for r in subset:
        key = (r["workload"], r["index"], r["frames"])
        best[key] = max(best.get(key, 0.0), float(r["hit_ratio"]))
    out = [f"<table><caption>{caption}</caption>",
           "<tr><th>Workload</th><th>Frames</th><th>Policy</th><th>Hits</th><th>Misses</th>"
           "<th>Ratio</th><th>WB</th></tr>"]
    prev = None
    for r in subset:
        key = (r["workload"], r["index"], r["frames"])
        sep = ' class="sep"' if prev is not None and key != prev else ""
        prev = key
        b = ' class="best"' if float(r["hit_ratio"]) == best[key] else ""
        out.append(f"<tr{sep}><td>{r['workload']}{INDEX[r['index']]}</td><td>{r['frames']}</td>"
                   f"<td>{LABEL[r['policy']]}</td><td>{int(r['hits']):,}</td><td>{int(r['misses']):,}</td>"
                   f"<td{b}>{r['hit_ratio']}</td><td>{int(r['writebacks']):,}</td></tr>")
    out.append("</table>")
    return "\n".join(out)


assert len(rows) == 48, len(rows)
left = table(rows[:24], "Table 1a. Buffer-pool traces (24 runs)")
right = table(rows[24:], "Table 1b. Index workloads (24 runs)")
tables = (f'<div class="tables">{left}\n{right}</div>\n'
          '<p class="note">Ratio = hit ratio, best in each group in bold. WB = write-backs; they are 0 on '
          '<code>zipf_reads</code> and <code>scan_pollution</code> because they contain only reads.</p>')

src = open(SRC).read()
html = src.replace("<!--RESULTS_TABLE-->", tables).replace("<!--TEAM-->", team)
open(HTML, "w").write(html)
print("wrote", HTML)

chrome = shutil.which("google-chrome") or shutil.which("chromium")
mac = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
if not chrome and os.path.exists(mac):
    chrome = mac
if chrome:
    subprocess.run([chrome, "--headless", "--disable-gpu", "--no-pdf-header-footer",
                    "--allow-file-access-from-files", f"--print-to-pdf={PDF}", "file://" + HTML],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    print("wrote", PDF)
else:
    print("Chrome not found: open report/report.html and print it to PDF")
