"""Build report/Home_Appliances_Control_Report.pdf from report/sections/*.md.

Run from anywhere:  python report/build_report.py
Needs Python 3 (standard library only) and Google Chrome or Microsoft Edge.

Conventions in the section files:
- "**Table N.** text" on the line before a table  -> caption ABOVE the table.
- "**Figure N.** text" on the line after an image -> caption BELOW the figure.
The build stops if a table or a figure has no caption, or if the numbers are
not 1, 2, 3 ... in reading order. The contents page and the lists of figures
and tables are generated; their page numbers are read back from the PDF, so
the document is printed twice.
"""
import html
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
OUT = ROOT / "Home_Appliances_Control_Report.pdf"
ORDER = ["overview", "contributions", "flowcharts", "components",
         "wiring", "photos", "problems"]
TEAM = [("Abdelrahman Sherif Medhat", "2300100"),
        ("Zeyad Osama Mohamed", "2300678"),
        ("Omar Ashraf Abdelhamed", "2301056"),
        ("Omar Khaled Abdelaty", "2300366"),
        ("Omar Ahmed Hassan", "2300206")]
BROWSERS = [r"C:\Program Files\Google\Chrome\Application\chrome.exe",
            r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"]

CSS = """
@page { size: A4; margin: 24mm 22mm 22mm 25mm;
  @bottom-center { content: counter(page); font: 10pt 'Times New Roman'; } }
@page :first { @bottom-center { content: none; } }
* { box-sizing: border-box; }
body { font: 11.5pt/1.42 'Times New Roman', serif; color: #000; margin: 0; }
p, li { text-align: justify; hyphens: auto; }
p { margin: 0 0 8pt; orphans: 3; widows: 3; }
ul { margin: 0 0 9pt; padding-left: 18pt; } li { margin-bottom: 3pt; }
h1, h2 { font-family: 'Times New Roman', serif; color: #12305f; text-align: left;
  break-after: avoid; line-height: 1.2; }
h1 { font-size: 17pt; margin: 20pt 0 9pt; border-bottom: 1pt solid #12305f; padding-bottom: 3pt; }
h2 { font-size: 13pt; margin: 13pt 0 6pt; }
code { font: 0.84em Consolas, monospace; overflow-wrap: anywhere; hyphens: none; }
h1 code, h2 code { font-size: 0.88em; }
a { color: #12305f; text-decoration: none; }
table { width: 100%; border-collapse: collapse; margin: 6pt 0 13pt; font-size: 9.6pt; line-height: 1.28; }
caption { caption-side: top; text-align: center; font-size: 10.5pt; padding: 0 0 5pt; break-after: avoid; }
th, td { border: 0.6pt solid #8a94a6; padding: 3pt 5pt; text-align: left; vertical-align: top; hyphens: auto; }
th { background: #e6ebf4; hyphens: manual; }
thead { display: table-header-group; } tr { break-inside: avoid; }
td.num, th.num { text-align: right; white-space: nowrap; }
.nw { white-space: nowrap; }
figure { margin: 8pt 0 13pt; text-align: center; break-inside: avoid; }
figure img { max-width: 100%; max-height: 158mm; }
figcaption { font-size: 10.5pt; text-align: center; margin-top: 5pt; }
.photos { display: grid; grid-template-columns: repeat(3, 1fr); gap: 4mm 6mm; }
.photos figure { margin: 0; } .photos img { width: 100%; border: 0.5pt solid #8a94a6; }
.cover { height: 245mm; text-align: center; display: flex; flex-direction: column; align-items: center; }
.cover p { text-align: center; hyphens: none; margin: 0 0 4pt; }
.cover .uni { font-size: 15pt; margin-top: 10mm; }
.cover .title { font-size: 28pt; font-weight: bold; color: #12305f; margin: 42mm 0 6pt; }
.cover .kind { font-size: 17pt; } .cover .hw { margin-top: 5mm; font-size: 12.5pt; }
.cover .by { margin-top: 32mm; font-weight: bold; font-size: 13pt; }
.team { width: auto; margin: 4pt auto; font-size: 12.5pt; } .team td { border: 0; padding: 2.5pt 14pt; }
.cover .date { margin-top: auto; }
.front { break-before: page; } .front h1 { margin-top: 0; }
.lists h1:not(:first-child) { margin-top: 18pt; }
.toc { display: flex; align-items: baseline; margin: 0 0 3.5pt; }
.toc.l1 { font-weight: bold; margin-top: 7pt; } .toc.l2 { padding-left: 14pt; }
.toc i { flex: 1; border-bottom: 1pt dotted #555; margin: 0 5pt; min-width: 10pt; }
.toc a { color: #000; max-width: 88%; }
.body { break-before: page; } .body > h1:first-child { margin-top: 0; }
"""


def inline(text):
    """Markdown inline markup to HTML; code spans are protected first."""
    codes = []

    def keep(m):
        # allow a line break after / _ . ( inside long names
        c = html.escape(m.group(1), quote=False)
        codes.append("<code>" + re.sub(r"([/_(.|])(?=\w)", r"\1<wbr>", c) + "</code>")
        return "\x00%d\x00" % (len(codes) - 1)

    t = re.sub(r"`([^`]+)`", keep, text)
    t = html.escape(t, quote=False)
    t = re.sub(r"\[([^\]]+)\]\(([^)\s]+)\)", lambda m: '<a href="%s">%s</a>' % (m[2], m[1])
               if m[2].startswith("http") else m[0], t)
    t = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", t)
    # keep a number with its unit
    t = re.sub(r"(\d) (V|mV|ms|s|A|B|KB|kΩ|Ω|µF|nF|°C|MHz|Hz|baud|EGP)\b", "\\1\u00a0\\2", t)
    return re.sub("\x00(\\d+)\x00", lambda m: codes[int(m[1])], t)


class Doc:
    def __init__(self):
        self.out, self.heads, self.figs, self.tabs = [], [], [], []

    def anchor(self, kind, items, label):
        ident = "%s%d" % (kind, len(items) + 1)
        items.append((ident, label))
        return ident

    def table(self, rows, cap):
        if cap is None or cap[0] != "Table" or int(cap[1]) != len(self.tabs) + 1:
            sys.exit("table without the right caption (expected Table %d): %s"
                     % (len(self.tabs) + 1, rows[0]))
        ident = self.anchor("tab", self.tabs, cap[2])
        cells = [[c.strip() for c in re.split(r"(?<!\\)\|", re.sub(
            r"`[^`]*`", lambda m: m[0].replace("|", "\x01"), r.strip()))[1:-1]] for r in rows]
        cells = [[c.replace("\x01", "|").replace("\\|", "|") for c in r] for r in cells]
        num = [bool(re.search(r"\((B|EGP)\)|^RAM", h)) and "B)" in h for h in cells[0]]
        nowrap = [h in ("Date", "Header", "#", "Qty") for h in cells[0]]

        def row(r, tag):
            o = "<tr>"
            for c, n, w in zip(r, num, nowrap):
                cls = ' class="num"' if n else ' class="nw"' if w else ""
                o += "<%s%s>%s</%s>" % (tag, cls, inline(c), tag)
            return o + "</tr>"
        self.out.append('<table id="%s"><caption><b>Table %s.</b> %s</caption><thead>%s</thead><tbody>%s</tbody></table>'
                        % (ident, cap[1], inline(cap[2]), row(cells[0], "th"),
                           "".join(row(r, "td") for r in cells[2:])))

    def figure(self, src, alt, cap):
        if cap is None or cap[0] != "Figure" or int(cap[1]) != len(self.figs) + 1:
            sys.exit("figure without the right caption (expected Figure %d): %s"
                     % (len(self.figs) + 1, src))
        path = (ROOT / "sections" / src).resolve()
        if not path.is_file():
            sys.exit("missing figure file: %s" % path)
        ident = self.anchor("fig", self.figs, cap[2])
        self.out.append('<figure id="%s"><img src="%s" alt="%s"><figcaption><b>Figure %s.</b> %s</figcaption></figure>'
                        % (ident, path.as_uri(), html.escape(alt), cap[1], inline(cap[2])))

    def section(self, text):
        text = re.sub(r"<!--.*?-->", "", text, flags=re.S)
        blocks = [b for b in re.split(r"\n\s*\n", text.strip()) if b.strip()]
        capre = re.compile(r"\*\*(Table|Figure) (\d+)\.\*\* (.+)$")
        pending, i, first_photo = None, 0, None
        while i < len(blocks):
            b = blocks[i].strip()
            m = re.match(r"(#{1,2}) (.+)$", b)
            img = re.match(r"!\[(.*?)\]\((.+?)\)$", b)
            if m:
                lvl = len(m[1])
                ident = "sec%d" % (len(self.heads) + 1)
                self.heads.append((ident, m[2], lvl))
                self.out.append('<h%d id="%s">%s</h%d>' % (lvl, ident, inline(m[2]), lvl))
            elif img:
                cap = capre.match(blocks[i + 1].strip()) if i + 1 < len(blocks) else None
                photo = "/photo_" in img[2]
                if photo and first_photo is None:
                    first_photo = len(self.out)
                    self.out.append('<div class="photos">')
                self.figure(img[2], img[1], cap.groups() if cap else None)
                i += 1
            elif capre.match(b):
                pending = capre.match(b).groups()
            elif b.startswith("|"):
                self.table(b.split("\n"), pending)
                pending = None
            elif b.startswith("- "):
                self.out.append("<ul>%s</ul>" % "".join(
                    "<li>%s</li>" % inline(x) for x in re.split(r"\n?^- ", b, flags=re.M) if x.strip()))
            else:
                self.out.append("<p>%s</p>" % inline(b.replace("\n", " ")))
            i += 1
        if first_photo is not None:
            self.out.append("</div>")


def toc_line(ident, label, pages, cls):
    return '<div class="toc %s"><a href="#%s">%s</a><i></i><span>%s</span></div>' % (
        cls, ident, inline(label), pages.get(ident, "0"))


def page_html(doc, pages):
    team = "".join("<tr><td>%s</td><td>%s</td></tr>" % m for m in TEAM)
    cover = ('<div class="cover"><p class="uni">Ain Shams University</p>'
             '<p style="font-size:13pt">Faculty of Engineering</p>'
             '<p style="font-size:13pt;margin-top:5mm">CSE322: Introduction to Embedded Systems</p>'
             '<p class="title">Home Appliances Control</p><p class="kind">Technical Report</p>'
             '<p class="hw">Bluetooth-controlled home prototype on the TM4C123GH6PM LaunchPad<br>with an Android app</p>'
             '<p class="by">Prepared by</p><table class="team">%s</table>'
             '<p class="date">Fall 2026</p></div>' % team)
    toc = '<div class="front"><h1>Table of Contents</h1>%s</div>' % "".join(
        toc_line(i, t, pages, "l%d" % l) for i, t, l in doc.heads)
    lists = '<div class="front lists"><h1>List of Figures</h1>%s<h1>List of Tables</h1>%s</div>' % (
        "".join(toc_line(i, "Figure %d. %s" % (n, t), pages, "") for n, (i, t) in enumerate(doc.figs, 1)),
        "".join(toc_line(i, "Table %d. %s" % (n, t), pages, "") for n, (i, t) in enumerate(doc.tabs, 1)))
    return ('<!doctype html><html lang="en"><head><meta charset="utf-8">'
            '<title>Home Appliances Control - Technical Report</title><style>%s</style></head><body>%s%s%s'
            '<div class="body">%s</div></body></html>' % (CSS, cover, toc, lists, "\n".join(doc.out)))


def print_pdf(browser, text, out, work):
    src = Path(work) / "report.html"
    src.write_text(text, encoding="utf-8")
    subprocess.run([browser, "--headless", "--disable-gpu", "--no-pdf-header-footer",
                    "--generate-pdf-document-outline", "--allow-file-access-from-files",
                    "--user-data-dir=" + os.path.join(work, "profile"),
                    "--print-to-pdf=" + str(out), src.as_uri()],
                   check=True, capture_output=True, timeout=120)


def read_pages(pdf):
    """Map every link target of the PDF to its page number."""
    d = pdf.read_bytes()
    objs = {int(m[1]): m[2] for m in re.finditer(rb"(?m)^(\d+) 0 obj\s(.*?)\sendobj", d, re.S)}
    order = []

    def walk(n):
        o = objs[n]
        if b"/Kids" in o:
            for k in re.findall(rb"(\d+) 0 R", re.search(rb"/Kids\s*\[(.*?)\]", o, re.S)[1]):
                walk(int(k))
        else:
            order.append(n)
    walk(int(re.search(rb"/Type\s*/Catalog.*?/Pages (\d+) 0 R|/Pages (\d+) 0 R.*?/Type\s*/Catalog", d, re.S).group(1)
             or re.search(rb"/Pages (\d+) 0 R", d)[1]))
    dests = re.findall(rb"/((?:sec|fig|tab)\d+)\s*\[(\d+) 0 R", d)
    return {k.decode(): str(order.index(int(p)) + 1) for k, p in dests}, len(order)


def main():
    browser = next((b for b in BROWSERS if os.path.isfile(b)), None)
    if browser is None:
        sys.exit("Chrome or Edge not found")
    doc = Doc()
    for name in ORDER:
        doc.section((ROOT / "sections" / (name + ".md")).read_text(encoding="utf-8"))
    wanted = {i for i, *_ in doc.heads + doc.figs + doc.tabs}
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as work:
        tmp = Path(work) / "out.pdf"
        pages = {}
        for _ in range(3):
            print_pdf(browser, page_html(doc, pages), tmp, work)
            new, count = read_pages(tmp)
            if wanted - set(new):
                sys.exit("no page found for: %s" % sorted(wanted - set(new)))
            if new == pages:
                break
            pages = new
        else:
            sys.exit("page numbers did not settle")
        OUT.write_bytes(tmp.read_bytes())
    print("%s: %d pages, %d figures, %d tables" % (OUT.name, count, len(doc.figs), len(doc.tabs)))


if __name__ == "__main__":
    main()
