import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

try:
    import markdown
except ImportError:
    sys.exit("markdown not found, install it with: python -m pip install markdown")

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
DOC_DIR = os.path.join(SCRIPT_DIR, "Assets", "BarelyMusician", "Documentation")

CHROME_NAMES = ["chrome", "chrome.exe", "google-chrome", "google-chrome-stable", "chromium"]
CHROME_PATHS = [
    os.path.join(os.environ.get("PROGRAMFILES", "C:/Program Files"), "Google/Chrome/Application/chrome.exe"),
    os.path.join(
        os.environ.get("PROGRAMFILES(X86)", "C:/Program Files (x86)"), "Google/Chrome/Application/chrome.exe"
    ),
    os.path.join(os.environ.get("LOCALAPPDATA", ""), "Google/Chrome/Application/chrome.exe"),
    "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
]

CSS = """
@page { size: A4; margin: 18mm 17mm 18mm 17mm; }
html { -webkit-print-color-adjust: exact; print-color-adjust: exact; }
body { font-family: 'Liberation Sans', Arial, sans-serif; font-size: 10pt; line-height: 1.5; color: #2b2b2b; }
h1, h2, h3 { color: #1f3d66; break-after: avoid; }
h1 { font-size: 22pt; margin: 0 0 12pt; padding-bottom: 6pt; border-bottom: 2px solid #1f3d66; }
h2 { font-size: 15pt; margin: 18pt 0 8pt; padding-bottom: 3pt; border-bottom: 1px solid #d5dde8; }
h3 { font-size: 11pt; margin: 14pt 0 6pt; }
p { margin: 0 0 8pt; orphans: 3; widows: 3; }
li { orphans: 3; widows: 3; margin-bottom: 3pt; }
a { color: #2a5b9c; }
code { font-family: 'Liberation Mono', Consolas, monospace; font-size: 8.5pt; background: #eef1f5; padding: 1px 3px; border-radius: 2px; }
pre { background: #f6f8fa; border-left: 4px solid #6f86a8; padding: 10pt 12pt; break-inside: avoid; font-size: 7.5pt; line-height: 1.35; }
pre code { background: none; padding: 0; font-size: 7.5pt; line-height: 1.35; }
ol, ul { margin: 0 0 8pt; padding-left: 24pt; }
.toc ul { list-style: none; padding-left: 0; margin: 0; }
.toc ul ul { padding-left: 16pt; }
.toc li { margin: 3pt 0; }
table { border-collapse: collapse; width: 100%; margin: 4pt 0 10pt; font-size: 9pt; }
tr { break-inside: avoid; }
th, td { border: 1px solid #d5dde8; padding: 4pt 6pt; text-align: left; vertical-align: top; }
th { background: #eef1f5; color: #1f3d66; }
"""


def parse_args():
    parser = argparse.ArgumentParser(
        description="generate the unity documentation pdf from its markdown",
        allow_abbrev=False,
    )
    parser.add_argument(
        "--input",
        default=os.path.join(DOC_DIR, "BarelyMusicianUnity.md"),
        help="specify the markdown file (defaults to the unity documentation)",
    )
    parser.add_argument(
        "--output",
        default=None,
        help="specify the pdf file (defaults to the input file with the pdf extension)",
    )
    parser.add_argument(
        "--chrome",
        default=None,
        help="specify the chrome executable (defaults to the one found in path or the default install location)",
    )
    return parser.parse_args()


def find_chrome(chrome):
    if chrome:
        path = chrome if os.path.isfile(chrome) else shutil.which(chrome)
        if not path:
            sys.exit(f"chrome not found at {chrome}")
        return path
    for name in CHROME_NAMES:
        path = shutil.which(name)
        if path:
            return path
    for path in CHROME_PATHS:
        if os.path.isfile(path):
            return path
    sys.exit("chrome not found, specify it with --chrome")


def slugify(value, separator):
    return re.sub(r"[^a-z0-9 -]", "", value.lower()).strip().replace(" ", separator)


def markdown_to_html(text):
    # Replace the table of contents with a "Contents" section without the title entry.
    lines = text.replace("\r\n", "\n").split("\n")
    toc_begin = next(i for i, line in enumerate(lines) if line.startswith("- [") and "](#" in line)
    toc_end = toc_begin
    while toc_end < len(lines) and lines[toc_end].strip().startswith("- ["):
        toc_end += 1
    toc = []
    for line in lines[toc_begin + 1 : toc_end]:
        indent = len(line) - len(line.lstrip())
        toc.append("    " * (indent // 2 - 1) + line.lstrip())
    lines[toc_begin:toc_end] = ["## Contents", "", '<div class="toc" markdown="1">', ""] + toc + ["", "</div>"]

    body = markdown.markdown(
        "\n".join(lines),
        extensions=["tables", "fenced_code", "toc", "md_in_html"],
        extension_configs={"toc": {"slugify": slugify}},
    )
    title = lines[0].lstrip("# ").strip()
    return (
        f'<!DOCTYPE html><html><head><meta charset="utf-8"><title>{title}</title>'
        f"<style>{CSS}</style></head><body>{body}</body></html>"
    )


def main():
    args = parse_args()
    input_path = os.path.abspath(args.input)
    output_path = os.path.abspath(args.output or os.path.splitext(input_path)[0] + ".pdf")
    chrome = find_chrome(args.chrome)

    with open(input_path, encoding="utf-8") as file:
        html = markdown_to_html(file.read())
    with tempfile.TemporaryDirectory() as temp_dir:
        html_path = os.path.join(temp_dir, "doc.html")
        with open(html_path, "w", encoding="utf-8") as file:
            file.write(html)
        subprocess.run(
            [
                chrome,
                "--headless=new",
                "--disable-gpu",
                "--no-pdf-header-footer",
                "--generate-pdf-document-outline",
                f"--print-to-pdf={output_path}",
                "file:///" + html_path.replace("\\", "/").lstrip("/"),
            ],
            check=True,
            capture_output=True,
        )
    print(f"Generated {output_path}")


if __name__ == "__main__":
    main()
