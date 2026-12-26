"""Embed item names and only documented planner source text for the C writer."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def generate(source=None, output=None, origins=None):
    source = Path(source or ROOT / "site/src/data/planner.json")
    output = Path(output or ROOT / "companion/build_items.h")
    # The public checkout has no planner data; its export carries the generated file.
    if not source.is_file() and output.is_file():
        return
    def literal(text):
        return '"' + ''.join('\\%03o' % b for b in text.encode("utf-8")) + '"'
    # One line per item from item-sources.py; the planner's own text covers the rest.
    origins = Path(origins or source.parent / "item-sources.json")
    known = json.loads(origins.read_text()) if origins.is_file() else {}
    rows = ["/* Generated from planner.json by build_items.py. */",
            "static const BuildItem sf_build_items[] = {"]
    for item in sorted(json.loads(source.read_text())["items"], key=lambda x: x["id"]):
        availability = item.get("availability", {})
        source_text = availability.get("text", "") if availability.get("status") == "source-known" else ""
        source_text = known.get(str(item["id"]), source_text)
        rows.append('{%d,%s,%s},' % (item["id"], literal(item["name"]), literal(source_text)))
    rows.append("};\n")
    output.write_text('\n'.join(rows), encoding="ascii")


if __name__ == "__main__":
    generate()
