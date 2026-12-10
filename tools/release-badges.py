"""Render the README badges from this repository's GitHub release metadata."""
import json
import os
from pathlib import Path
import subprocess
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
REPO = os.environ.get("GITHUB_REPOSITORY", "ievy3/Peel-3DS")


def api(endpoint, *, pages=False):
    args = ["gh", "api", f"repos/{REPO}/{endpoint}"]
    if pages:
        args.extend(["--paginate", "--slurp"])
    return json.loads(subprocess.check_output(args))


def badge(filename, label, value, color):
    # Reserve room for both fields, including tags longer than a typical version.
    left = 12 + 7 * len(label)
    width = left + 12 + 7 * len(value)
    description = f"{label}: {value}"
    svg = ET.Element("svg", xmlns="http://www.w3.org/2000/svg", width=str(width),
                     height="20", role="img", attrib={"aria-label": description})
    ET.SubElement(svg, "title").text = description
    clip = ET.SubElement(ET.SubElement(svg, "defs"), "clipPath", id="edges")
    ET.SubElement(clip, "rect", width=str(width), height="20", rx="3")
    bars = ET.SubElement(svg, "g", attrib={"clip-path": "url(#edges)"})
    ET.SubElement(bars, "rect", width=str(left), height="20", fill="#555")
    ET.SubElement(bars, "rect", x=str(left), width=str(width-left), height="20", fill=color)
    text = ET.SubElement(svg, "g", fill="white", attrib={
        "font-family": "Verdana,DejaVu Sans,sans-serif", "font-size": "11", "text-anchor": "middle"})
    for caption, center in [(label, left / 2), (value, (left + width) / 2)]:
        ET.SubElement(text, "text", x=str(center), y="14").text = caption
    ET.indent(svg)
    (ROOT / "assets" / filename).write_bytes(ET.tostring(svg, encoding="utf-8") + b"\n")


def main():
    releases = [r for page in api("releases?per_page=100", pages=True)
                for r in page if not r["draft"]]
    has_stable = any(not r["prerelease"] for r in releases)
    version = api("releases/latest")["tag_name"] if has_stable else "Unreleased"
    total = sum(asset["download_count"] for r in releases
                for page in api(f"releases/{r['id']}/assets?per_page=100", pages=True)
                for asset in page)
    badge("current-release.svg", "Current Release", version, "#167645" if has_stable else "#626d78")
    badge("github-downloads.svg", "GitHub Downloads", f"{total:,}", "#176da3")


if __name__ == "__main__":
    main()
