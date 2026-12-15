#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build the PDF user guide from docs/user-guide/chapters/*.md.

    python3 tools/build_user_guide.py [--snapshots BUILD_DIR] [-o OUT.pdf]

Needs pandoc and WeasyPrint (sudo apt install pandoc weasyprint, or
pip install weasyprint). Chapters are joined in file-name order. These
placeholders are filled in from the source, so they stay current:

    {{VERSION}} {{DATE}}   from app-builder.json and today's date
    {{MORSE_CHART}}        letters, numbers and punctuation, from
                           src/core/morse_table.cpp
    {{PROSIGNS}}           prosigns, from the same table
    {{HAM_WORDS}}          data/words/ham.txt

--snapshots BUILD_DIR re-renders the screenshots in docs/user-guide/images
with BUILD_DIR/cardputer-morse --snapshot (a desktop build).
"""
import argparse
import datetime
import html
import json
import re
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GUIDE = ROOT / "docs" / "user-guide"

# Screenshot name -> --snapshot screen name. decodenow.png is a photo of a
# live decode and is not rendered here.
SNAPSHOTS = ["home", "learn", "practice", "listen", "send", "decode", "settings", "freekey", "about",
             "lessons", "progress", "copy", "hearpress", "newchar", "sendpractice",
             "potaqso", "potacopy", "fist", "qso", "sprint", "lists", "settingsound", "bluetooth", "station", "exchanges"]


def morse_table():
    src = (ROOT / "src" / "core" / "morse_table.cpp").read_text()
    rows = re.findall(r'\{"((?:\\"|[^"])+)",\s*"([.-]+)",\s*"[^"]*",\s*"([^"]*)"\}', src)
    return [(sym.replace('\\"', '"'), pat, name) for sym, pat, name in rows]


def html_table(cls, header, rows, cell_classes=None):
    out = [f'<table class="{cls}"><thead><tr>']
    out += [f"<th>{html.escape(h)}</th>" for h in header]
    out.append("</tr></thead><tbody>")
    for r in rows:
        out.append("<tr>")
        for i, c in enumerate(r):
            k = cell_classes[i % len(cell_classes)] if cell_classes else ""
            out.append(f'<td class="{k}">{html.escape(c)}</td>')
        out.append("</tr>")
    out.append("</tbody></table>")
    return "".join(out)


def side_by_side(items, per_row, header, classes):
    """Lay (a, b, c) items out in `per_row` column groups to save pages."""
    n = (len(items) + per_row - 1) // per_row
    rows = []
    for i in range(n):
        row = []
        for g in range(per_row):
            k = g * n + i
            row += list(items[k]) if k < len(items) else [""] * len(header)
        rows.append(row)
    return html_table("chart", header * per_row, rows, classes * per_row)


def chart_and_prosigns():
    table = morse_table()
    pattern = lambda p: p.replace(".", "·").replace("-", "–")
    chars = [(s, pattern(p), n) for s, p, n in table if not s.startswith("<")]
    pros = [(s.strip("<>"), pattern(p), n) for s, p, n in table if s.startswith("<")]
    # Prosign meanings come from the spoken name: "A R, end of message".
    src = (ROOT / "src" / "core" / "morse_table.cpp").read_text()
    meaning = dict(re.findall(r'\{"<(\w+)>",\s*"[.-]+",\s*"[^,"]*,\s*([^"]*)"', src))
    pros = [(s, p, meaning.get(s, n).capitalize()) for s, p, n in pros]
    return (side_by_side(chars, 2, ["", "Code", "Phonetic"], ["ch", "pat", ""]),
            html_table("chart", ["Prosign", "Code", "Meaning"], pros, ["ch", "pat", ""]))


def ham_words():
    items = []
    for line in (ROOT / "data" / "words" / "ham.txt").read_text().splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        word, _, spoken = line.partition("|")
        items.append((word, spoken))
    n = (len(items) + 1) // 2
    rows = []
    for i in range(n):
        r = list(items[i])
        r += list(items[i + n]) if i + n < len(items) else ["", ""]
        rows.append(r)
    return html_table("words", ["Sent", "Spoken", "Sent", "Spoken"], rows, ["ch", "", "ch", ""])


def ppm_to_png(ppm: Path, png: Path, scale=2):
    data = ppm.read_bytes()
    parts = data.split(maxsplit=4)
    w, h = int(parts[1]), int(parts[2])
    px = parts[4][: w * h * 3]
    raw = bytearray()
    for y in range(h):
        row = px[y * w * 3:(y + 1) * w * 3]
        wide = b"".join(row[x * 3:x * 3 + 3] * scale for x in range(w))
        raw += (b"\0" + wide) * scale

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    png.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w * scale, h * scale, 8, 2, 0, 0, 0))
                    + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))


def render_snapshots(build: Path):
    exe = build / "cardputer-morse"
    with tempfile.TemporaryDirectory() as tmp:
        for name in SNAPSHOTS:
            ppm = Path(tmp) / f"{name}.ppm"
            subprocess.run([str(exe), "--snapshot", name, str(ppm)], cwd=ROOT, check=True,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            ppm_to_png(ppm, GUIDE / "images" / f"{name}.png")
            print(f"  images/{name}.png")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-o", "--output", default=str(ROOT / "dist" / "cardputer-morse-user-guide.pdf"))
    ap.add_argument("--snapshots", metavar="BUILD_DIR", help="re-render screenshots from a desktop build")
    ap.add_argument("--html", action="store_true", help="also keep the intermediate HTML next to the PDF")
    args = ap.parse_args()

    if args.snapshots:
        render_snapshots(Path(args.snapshots).resolve())

    version = json.loads((ROOT / "app-builder.json").read_text())["version"]
    chart, prosigns = chart_and_prosigns()
    fill = {
        "VERSION": version,
        "DATE": datetime.date.today().strftime("%B %Y"),
        "MORSE_CHART": chart,
        "PROSIGNS": prosigns,
        "HAM_WORDS": ham_words(),
    }

    def subst(text):
        return re.sub(r"\{\{(\w+)\}\}", lambda m: fill.get(m.group(1), m.group(0)), text)

    chapters = sorted((GUIDE / "chapters").glob("*.md"))
    md = "\n\n".join(subst(p.read_text()) for p in chapters)
    out = Path(args.output).resolve()
    out.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as tmp:
        cover = Path(tmp) / "cover.html"
        cover.write_text(subst((GUIDE / "cover.html").read_text()))
        page = Path(tmp) / "guide.html"
        subprocess.run(
            ["pandoc", "-f", "markdown", "-t", "html5", "--standalone", "--toc", "--toc-depth=2",
             "--metadata", f"title=Cardputer Morse user guide {version}", "--variable", "pagetitle=Cardputer Morse",
             "--include-before-body", str(cover), "--css", str(GUIDE / "guide.css"), "-o", str(page)],
            input=md, text=True, check=True)
        # Pandoc adds its own title block and default styles; the cover
        # replaces the first, guide.css the second.
        text = page.read_text()
        text = re.sub(r'<header id="title-block-header">.*?</header>', "", text, flags=re.S)
        text = re.sub(r"<style>.*?</style>", "", text, flags=re.S)
        # Let tables size their columns to their content.
        text = re.sub(r"<colgroup>.*?</colgroup>", "", text, flags=re.S)
        page.write_text(text)
        if args.html:
            out.with_suffix(".html").write_text(text)
        from weasyprint import HTML  # imported late so --help works without it
        HTML(filename=str(page), base_url=str(GUIDE)).write_pdf(str(out))
    print(out)


if __name__ == "__main__":
    sys.exit(main())
