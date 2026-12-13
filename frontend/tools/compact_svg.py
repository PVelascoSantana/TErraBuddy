#!/usr/bin/env python3
"""Compact SVG build assets while checking that their parsed contents are unchanged."""

import re
import sys
from pathlib import Path
from xml.etree import ElementTree


def signature(element):
    return (
        element.tag,
        element.attrib,
        (element.text or "").strip(),
        tuple(signature(child) for child in element),
    )


def main(source, target):
    original = Path(source).read_text(encoding="utf-8")
    # Whitespace-only SVG text nodes can be significant; leave such assets alone.
    if re.search(r"<(?:text|tspan|foreignObject)\b", original):
        compact = original
    else:
        compact = re.sub(r">\s+<", "><", original).strip()
    if signature(ElementTree.fromstring(original)) != signature(ElementTree.fromstring(compact)):
        raise ValueError(f"SVG changed semantically: {source}")
    Path(target).write_text(compact, encoding="utf-8")


if __name__ == "__main__":
    main(*sys.argv[1:])
