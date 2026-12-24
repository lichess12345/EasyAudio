#!/usr/bin/env python3
"""Build docs/EasyAudio-Lite-Manual.pdf from docs/MANUAL.md + docs/img + the parameter list.

Usage: python3 docs/build_manual.py <path to ClaritySnapshot binary>
Needs pandoc and wkhtmltopdf. Without them (Windows): the GitHub CLI turns the Markdown into HTML and Chrome or Edge prints it. Writes docs/PARAMETERS.md and docs/EasyAudio-Lite-Manual.pdf.
"""
import html, json, os, re, shutil, subprocess, sys
from pathlib import Path

DOCS = Path(__file__).resolve().parent

GROUPS = [  # (title, id regex) - first match wins
    ("Monitor and global", r"^(bypass|delta|abMatch|liveMode|resolution|osLive|osRender|input|output|wet|clipOn|clipCeiling|ioLink|autoGain|cleanOn|enhanceOn|motionOn|satOn)$"),
    ("CLEAN", r"^(strength|detail|attack|release|bright|harmonic|percussive|knee|transient|resDepth|resSelectivity|resThreshold|range|mix|cleanMasking|cleanHoleFill|earModel|node\d.*)$"),
    ("DE-CLICK", r"^declick"),
    ("RESYNTHESIS", r"^(sub|subNote|lowHarm|midHarm|highHarm|enhMode|harm(Low|Mid|High)Hz|harmColor|air|airBand.*)$"),
    ("MOTION", r"^(motionRate|xover[123]|b\d.*)$"),
    ("Band filters", r"^(xoverMode|xoverMixHz|xoverSlope)$"),
    ("SHAPER - focus, punch, dynamics (per band)", r"^s\d(Dyn.*|Harm|TrAtk|TrSus|TrFocus|TrLen|TrSoft|MS|TS)$"),
    ("SHAPER - band split, saturation, output", r"^(shXover\d|s\d.*)$"),
    ("ANALYZER - stereo and M/S EQ", r"^(mono.*|bassAudition|widthAbove|balance|stereoOn|midVolume|sideVolume|eq.*)$"),
]


def param_table(snapshot: str) -> str:
    rows = subprocess.run([snapshot, "--params"], capture_output=True, text=True, encoding="utf-8", check=True).stdout.splitlines()
    groups = {g: [] for g, _ in GROUPS}
    other = []
    for line in rows:
        pid, name, rng, dflt = (line.split("\t") + ["", "", "", ""])[:4]
        target = next((g for g, rx in GROUPS if re.search(rx, pid)), None)
        (groups[target] if target else other).append((name, rng, dflt, pid))
    out = []
    for g, items in list(groups.items()) + [("Other", other)]:
        if not items:
            continue
        out.append(f"\n## {g}\n\n| Name | Range / choices | Default | ID |\n|---|---|---|---|")
        for name, rng, dflt, pid in items:
            cell = lambda t: t.replace("|", "/")
            out.append(f"| {cell(name)} | {cell(rng)} | {cell(dflt)} | `{pid}` |")
    return "\n".join(out) + "\n"


CSS = """
@page { size: A4; margin: 16mm 15mm 18mm 15mm; }
html, body { max-width: none !important; margin: 0 !important; padding: 0 6px !important; }
body { font-family: 'DejaVu Sans', Arial, sans-serif; font-size: 10.5pt; line-height: 1.45; color: #1b2330; }
h1 { color: #0f8f86; font-size: 19pt; border-bottom: 2px solid #2fd3c4; padding-bottom: 3px; margin-top: 26px; page-break-after: avoid; }
h2 { color: #145c7a; font-size: 13.5pt; margin-top: 18px; page-break-after: avoid; }
.keep { page-break-inside: avoid; }
table { border-collapse: collapse; width: 100%; margin: 8px 0 12px; font-size: 9.3pt; page-break-inside: auto; }
tr { page-break-inside: avoid; }
th { background: #13202e; color: #fff; text-align: left; padding: 4px 6px; }
td { border-bottom: 1px solid #d5dde6; padding: 3px 6px; vertical-align: top; }
code { font-family: 'DejaVu Sans Mono', monospace; font-size: 8.8pt; background: #eef3f7; padding: 0 2px; }
pre { background: #13202e; color: #d9fffb; padding: 8px 10px; border-radius: 4px; font-size: 8.8pt; white-space: pre-wrap; }
pre code { background: none; color: inherit; }
figure { margin: 10px 0 14px; text-align: center; page-break-inside: avoid; }
img { max-width: 100%; border: 1px solid #2b3a4a; border-radius: 4px; }
figcaption { font-size: 8.8pt; color: #5b6b7b; margin-top: 3px; }
.cover { text-align: center; padding-top: 70mm; page-break-after: always; }
.cover h1 { border: none; font-size: 34pt; color: #13202e; margin: 0; }
.cover .xl { color: #2fd3c4; }
.cover p { font-size: 13pt; color: #456; }
#TOC { page-break-after: always; }
#TOC ul { list-style: none; padding-left: 14px; }
#TOC > ul { padding-left: 0; }
#TOC a { color: #13202e; text-decoration: none; }
"""


def add_page_numbers(pdf: Path, version: str):
    """Footer 'EasyAudio <version> - page n / N' on every page except the cover (wkhtmltopdf footers need patched Qt)."""
    import io
    from pypdf import PdfReader, PdfWriter, Transformation
    from reportlab.pdfgen import canvas
    reader = PdfReader(str(pdf)); writer = PdfWriter(); n = len(reader.pages)
    for i, src in enumerate(reader.pages):
        page = writer.add_page(src)   # pypdf 7: only pages of a writer can be merged into
        if i > 0:
            w, h = float(page.mediabox.width), float(page.mediabox.height)
            buf = io.BytesIO(); c = canvas.Canvas(buf, pagesize=(w, h + 18)); c.translate(0, 18)   # the footer gets a strip of its own below the text
            c.setFont("Helvetica", 8); c.setFillGray(0.45)
            c.drawCentredString(w / 2, -6, f"EasyAudio Lite {version}  -  page {i + 1} / {n}")
            c.save(); buf.seek(0)
            footer = PdfReader(buf).pages[0]
            page.merge_transformed_page(footer, Transformation().translate(0, -18), over=True, expand=False)
            for box in (page.mediabox, page.cropbox):
                box.lower_left = (0, -18)
    writer.add_metadata({"/Title": f"EasyAudio Lite {version} - User Manual", "/Author": "EasyAudio contributors"})
    with open(pdf, "wb") as f:
        writer.write(f)


def build_without_pandoc(full: str, cover: str, version: str, pdf: Path):
    """Same document through `gh api markdown` and a headless Chromium browser."""
    text = re.sub(r"^---[\s\S]*?---\n", "", full, count=1)
    text = re.sub(r"^!\[(.*)\]\((.*)\)$", r'<figure><img src="\2"><figcaption>\1</figcaption></figure>', text, flags=re.M)
    # GitHub drops relative image paths, so pictures travel as placeholders
    figures = re.findall(r"<figure>.*?</figure>", text)
    for i, f in enumerate(figures):
        text = text.replace(f, f"FIGURE-{i}-PLACEHOLDER", 1)
    body = subprocess.run(["gh", "api", "markdown", "--input", "-"], input=json.dumps({"text": text, "mode": "markdown"}),
                          capture_output=True, text=True, encoding="utf-8", check=True).stdout
    for i, f in enumerate(figures):
        body = body.replace(f"<p>FIGURE-{i}-PLACEHOLDER</p>", f).replace(f"<p dir=\"auto\">FIGURE-{i}-PLACEHOLDER</p>", f)
    if "PLACEHOLDER" in body:
        sys.exit("a picture did not find its place")
    toc = []
    def heading(m):
        level, title = m.group(1), re.sub(r"<[^>]+>", "", m.group(2)).strip()
        toc.append(f'<li style="margin-left:{16 * (int(level) - 1)}px"><a href="#s{len(toc)}">{title}</a></li>')
        return f'<h{level} id="s{len(toc) - 1}">{title}</h{level}>'
    body = re.sub(r"<div[^>]*class=\"markdown-heading\"[^>]*>|(?<=</a>)</div>", "", body)
    body = re.sub(r"<h([12])[^>]*>([\s\S]*?)</h\1>(?:<a [\s\S]*?</a>)?", heading, body)
    footer = (f'@page {{ @bottom-center {{ content: "EasyAudio Lite {version}  -  page " counter(page) " / " counter(pages); '
              'font: 8pt Arial; color: #777; } } @page :first { @bottom-center { content: ""; } }')
    page = DOCS / "_manual.html"
    page.write_text(f'<!DOCTYPE html><html><head><meta charset="utf-8"><title>EasyAudio Lite {version} - User Manual</title>'
                    f'<style>{CSS}{footer}</style></head><body>{cover}<nav id="TOC"><ul>{"".join(toc)}</ul></nav>{body}</body></html>', encoding="utf-8")
    places = [os.environ.get(v, "") + p for v in ("ProgramFiles", "ProgramFiles(x86)")
              for p in (r"\Google\Chrome\Application\chrome.exe", r"\Microsoft\Edge\Application\msedge.exe")]
    browser = next((b for b in places if Path(b).is_file()), None) or shutil.which("chromium") or sys.exit("no Chromium browser found")
    import tempfile
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:   # own profile: never touches an open browser
        subprocess.run([browser, "--headless", "--disable-gpu", f"--user-data-dir={profile}", "--no-pdf-header-footer",
                        "--allow-file-access-from-files", f"--print-to-pdf={pdf}", page.as_uri()], check=True, capture_output=True, timeout=120)
    page.unlink()


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    params = param_table(sys.argv[1])
    (DOCS / "PARAMETERS.md").write_text("# EasyAudio Lite - all parameters\n\nGenerated by `docs/build_manual.py` "
                                        "from the plugin itself (`ClaritySnapshot --params`).\n" + params, encoding="utf-8")
    md = (DOCS / "MANUAL.md").read_text(encoding="utf-8")
    version = re.search(r'version:\s*"([^"]+)"', md).group(1)
    full = md + params.replace("\n## ", "\n## A. ")
    cover = (f'<div class="cover"><h1>EASY<span class="xl">AUDIO</span> LITE</h1>'
             f'<p>User Manual - version {html.escape(version)}</p>'
             f'<p>Restoration and mastering plugin for AI-generated and codec-damaged audio<br>VST3 / CLAP / Standalone - '
             f'Windows, macOS, Linux</p><p>github.com/lichess12345/EasyAudio</p></div>')
    pdf = DOCS / "EasyAudio-Lite-Manual.pdf"
    if not (shutil.which("pandoc") and shutil.which("wkhtmltopdf")):
        build_without_pandoc(full, cover, version, pdf)
        print(f"wrote {pdf} and {DOCS / 'PARAMETERS.md'}")
        return
    tmp_md = DOCS / "_manual_full.md"
    tmp_html = DOCS / "_manual.html"
    tmp_md.write_text(full, encoding="utf-8")
    body = subprocess.run(["pandoc", str(tmp_md), "-f", "markdown", "-t", "html5", "--toc", "--toc-depth=2",
                           "-s",
                           "--metadata", "pagetitle=EasyAudio Lite Manual"],
                          capture_output=True, text=True, check=True, cwd=DOCS).stdout
    body = re.sub(r"<header[\s\S]*?</header>", cover, body, count=1)   # pandoc title block -> cover page
    body = body.replace("</head>", f"<style>{CSS}</style></head>", 1)
    # wkhtmltopdf ignores "page-break-after: avoid": keep headings on the page of what follows them
    body = re.sub(r"((?:<h[12][^>]*>(?:(?!</h[12]>)[\s\S])*</h[12]>\s*)+(?:<figure>[\s\S]*?</figure>|<p>[\s\S]*?</p>|<pre>[\s\S]*?</pre>))",
                  r'<div style="page-break-inside: avoid">\1</div>', body)
    tmp_html.write_text(body, encoding="utf-8")
    subprocess.run(["wkhtmltopdf", "--quiet", "--enable-local-file-access", "-s", "A4", "-B", "18mm",
                    "--footer-center", "EasyAudio Lite " + version + "  -  page [page] / [topage]", "--footer-font-size", "8",
                    "--footer-spacing", "4", str(tmp_html), str(pdf)], check=True, cwd=DOCS)
    tmp_md.unlink(); tmp_html.unlink()
    add_page_numbers(pdf, version)
    print(f"wrote {pdf} and {DOCS / 'PARAMETERS.md'}")


if __name__ == "__main__":
    main()
